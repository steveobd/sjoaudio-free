#include "core/Decibels.h"
#include "core/OptoCell.h"
#include "core/OptoCompressor.h"
#include "core/TubeAmplifier.h"

#include <array>
#include <cstdio>
#include <limits>
#include <numbers>
#include <string>
#include <vector>

namespace
{
constexpr double kSampleRate = 96000.0;
constexpr double kTone = 1000.0;

int failures = 0;

void report (bool ok, const std::string& what, const std::string& detail)
{
    std::printf ("%s  %s: %s\n", ok ? "ok  " : "FAIL", what.c_str(), detail.c_str());
    failures += ok ? 0 : 1;
}

void expectNear (const std::string& what, double actual, double expected, double tolerance)
{
    report (std::abs (actual - expected) <= tolerance, what,  // False for NaN.
            std::to_string (actual) + " (expected " + std::to_string (expected) + " +/- " + std::to_string (tolerance) + ")");
}

void expectBetween (const std::string& what, double actual, double low, double high)
{
    report (actual >= low && actual <= high, what,
            std::to_string (actual) + " (expected " + std::to_string (low) + " to " + std::to_string (high) + ")");
}

std::string whole (double value) { return std::to_string (static_cast<int> (value)); }

std::unique_ptr<ICompressor> make (const CompressorSettings& s)
{
    auto c = std::make_unique<OptoCompressor> (std::make_unique<OptoCell>(), std::make_unique<TubeAmplifier>());
    c->setSettings (s);
    c->prepare (kSampleRate, 1, 2);
    return c;
}

float feed (ICompressor& c, float sample)
{
    float* channels[] { &sample };
    c.process (channels, 1, 1);
    return sample;
}

float sine (double frequency, float levelDb, int i)
{
    return dbToGain (levelDb) * static_cast<float> (std::sin (2.0 * std::numbers::pi * frequency * i / kSampleRate));
}

void feedSine (ICompressor& c, double frequency, float levelDb, double seconds)
{
    for (int i = 0; i < static_cast<int> (seconds * kSampleRate); ++i)
        feed (c, sine (frequency, levelDb, i));
}

// Amplitudes of harmonics 0 (DC) to 11 over one second. Use whole-number frequencies.
using Harmonics = std::array<double, 12>;

Harmonics harmonics (ICompressor& c, double frequency, float levelDb, double settleSeconds = 4.0)
{
    feedSine (c, frequency, levelDb, settleSeconds);

    Harmonics re {}, im {}, result {};
    const auto total = static_cast<int> (kSampleRate);
    for (int i = 0; i < total; ++i)
    {
        const auto phase = 2.0 * std::numbers::pi * frequency * i / kSampleRate;
        const auto out = feed (c, sine (frequency, levelDb, i));
        for (size_t h = 0; h < re.size(); ++h)
        {
            re[h] += out * std::cos (static_cast<double> (h) * phase);
            im[h] += out * std::sin (static_cast<double> (h) * phase);
        }
    }
    for (size_t h = 0; h < re.size(); ++h)
        result[h] = std::hypot (re[h], im[h]) * (h == 0 ? 1.0 : 2.0) / total;
    return result;
}

double toDb (double gain) { return 20.0 * std::log10 (gain); }

double distortionPercent (const Harmonics& h)
{
    auto sum = 0.0;
    for (size_t i = 2; i < h.size(); ++i)
        sum += h[i] * h[i];
    return 100.0 * std::sqrt (sum) / h[1];
}

// Averaged over a cycle, because the reduction ripples a little with the wave.
float averageReductionDb (ICompressor& c, double frequency, float levelDb)
{
    const auto cycle = static_cast<int> (kSampleRate / frequency);
    auto sum = 0.0f;
    for (int i = 0; i < cycle; ++i)
    {
        feed (c, sine (frequency, levelDb, i));
        sum += c.getGainReductionDb();
    }
    return sum / static_cast<float> (cycle);
}

float settledReductionDb (const CompressorSettings& s, float levelDb)
{
    const auto c = make (s);
    feedSine (*c, kTone, levelDb, 1.0);
    return averageReductionDb (*c, kTone, levelDb);
}

// Turns Peak Reduction up until the tone settles at the given gain reduction.
CompressorSettings settingsForReduction (float reductionDb, float levelDb)
{
    CompressorSettings low, high;
    high.peakReduction = 1.0f;
    for (int i = 0; i < 12; ++i)
    {
        auto middle = low;
        middle.peakReduction = 0.5f * (low.peakReduction + high.peakReduction);
        (settledReductionDb (middle, levelDb) > reductionDb ? high : low) = middle;
    }
    return low;
}

// The expected figures in this file were measured on a reference compressor, with full scale as 0 dB.
void testStaticCurves()
{
    for (const auto levelDb : { 0.0f, 24.0f })
        expectNear ("Peak Reduction at 0 never compresses, tone at " + whole (levelDb) + " dBFS, dB", settledReductionDb ({}, levelDb), 0.0, 1.0e-6);

    constexpr std::array levels { -20.0f, -14.0f, -8.0f, -2.0f };
    struct Reference { Mode mode; float peakReduction; std::array<double, 4> reductionDb; };
    for (const auto& r : { Reference { Mode::compress, 0.292f, { 0.0, 0.0, 1.7, 6.0 } },
                           Reference { Mode::compress, 0.443f, { 0.2, 3.3, 7.9, 12.7 } },
                           Reference { Mode::compress, 0.564f, { 3.8, 8.5, 13.4, 18.2 } },
                           Reference { Mode::compress, 0.673f, { 8.6, 13.4, 18.3, 22.8 } },
                           Reference { Mode::limit, 0.292f, { 0.0, 0.0, 1.8, 6.2 } },
                           Reference { Mode::limit, 0.443f, { 0.2, 3.4, 8.2, 13.4 } },
                           Reference { Mode::limit, 0.564f, { 4.0, 8.9, 14.1, 19.5 } },
                           Reference { Mode::limit, 0.673f, { 8.9, 14.2, 19.6, 25.0 } } })
        for (size_t i = 0; i < levels.size(); ++i)
        {
            CompressorSettings s;
            s.mode = r.mode;
            s.peakReduction = r.peakReduction;
            expectNear (std::string (r.mode == Mode::compress ? "compress" : "limit") + ", Peak Reduction " + whole (100.0 * r.peakReduction + 0.5)
                            + ", tone at " + whole (levels[i]) + " dBFS, reduction dB",
                        settledReductionDb (s, levels[i]), r.reductionDb[i], 0.6);
        }
}

void testGain()
{
    CompressorSettings s;
    expectNear ("a quiet tone passes at unity gain, dB", toDb (harmonics (*make (s), kTone, -50.0f, 0.5)[1]), -50.0, 0.05);
    s.gainDb = 12.0f;
    expectNear ("gain is plain gain, dB", toDb (harmonics (*make (s), kTone, -50.0f, 0.5)[1]), -38.0, 0.05);
}

// A 1 kHz tone starts from silence, stops after a while, and the recovery is followed.
void testTiming()
{
    struct Point { double milliseconds, reductionDb; };
    struct Reference { double loudSeconds; std::array<Point, 3> attack; std::array<Point, 5> release; };

    constexpr float levelDb = -12.4f;
    CompressorSettings s;
    s.peakReduction = 0.564f;
    for (const auto& r : { Reference { 0.1, { { { 3.0, 7.4 }, { 10.0, 8.3 }, { 50.0, 9.4 } } },
                                       { { { 20.0, 7.0 }, { 40.0, 5.6 }, { 80.0, 3.9 }, { 300.0, 1.6 }, { 1200.0, 0.4 } } } },
                           Reference { 1.0, { { { 3.0, 7.4 }, { 10.0, 8.3 }, { 50.0, 9.4 } } },
                                       { { { 20.0, 8.0 }, { 40.0, 6.8 }, { 80.0, 5.3 }, { 300.0, 2.6 }, { 1200.0, 0.6 } } } } })
    {
        const auto c = make (s);
        const auto name = ", " + whole (1000.0 * r.loudSeconds) + " ms tone, reduction dB";
        const auto loudSamples = static_cast<int> (r.loudSeconds * kSampleRate);
        const auto toSamples = [] (double ms) { return static_cast<int> (ms * kSampleRate / 1000.0); };
        int i = 0;
        for (const auto& p : r.attack)
        {
            for (; i < toSamples (p.milliseconds); ++i)
                feed (*c, sine (kTone, levelDb, i));
            expectNear (whole (p.milliseconds) + " ms after the start" + name, c->getGainReductionDb(), p.reductionDb, 1.0);
        }
        for (; i < loudSamples; ++i)
            feed (*c, sine (kTone, levelDb, i));

        i = 0;
        for (const auto& p : r.release)
        {
            for (; i < toSamples (p.milliseconds); ++i)
                feed (*c, 0.0f);
            expectNear (whole (p.milliseconds) + " ms after the end" + name, c->getGainReductionDb(), p.reductionDb, 1.0);
        }
    }
}

// The reference compresses 6 dB more when treble joins a bass note of the same level. This one adds less, but much
// more than the 0 dB that following only the louder tone would give.
void testBassAndTrebleAddUp()
{
    constexpr float levelDb = -14.0f;
    CompressorSettings s;
    s.peakReduction = 0.564f;
    const auto reduction = [&] (float trebleShare)
    {
        const auto c = make (s);
        auto sum = 0.0f;
        const auto total = static_cast<int> (kSampleRate);
        for (int i = 0; i < 2 * total; ++i)
        {
            feed (*c, sine (60.0, levelDb, i) + trebleShare * sine (3000.0, levelDb, i));
            sum += i >= total ? c->getGainReductionDb() : 0.0f;
        }
        return sum / static_cast<float> (total);
    };
    expectBetween ("treble joining bass compresses more, dB added", reduction (1.0f) - reduction (0.0f), 2.5, 6.5);
}

void testUncompressedDistortion()
{
    struct Reference { float levelDb; double secondPercent, thirdPercent; };
    for (const auto& r : { Reference { -24.0f, 0.03, 0.0 }, Reference { -12.0f, 0.13, 0.0 }, Reference { -6.0f, 0.27, 0.02 },
                           Reference { 0.0f, 0.52, 0.16 } })
    {
        const auto h = harmonics (*make ({}), kTone, r.levelDb, 1.0);
        const auto name = "uncompressed tone at " + whole (r.levelDb) + " dBFS";
        expectNear (name + ", 2nd harmonic %", 100.0 * h[2] / h[1], r.secondPercent, 0.15);
        expectNear (name + ", 3rd harmonic %", 100.0 * h[3] / h[1], r.thirdPercent, 0.1);
        expectNear (name + ", no DC offset", h[0], 0.0, 1.0e-4);
    }
}

// The output stops rising near this level however hard it is driven.
void testCeiling()
{
    CompressorSettings s;
    s.gainDb = 18.0f;
    expectNear ("ceiling with 18 dB of gain on a full-scale tone, dBFS", toDb (harmonics (*make (s), kTone, 0.0f, 1.0)[1]), 7.5, 0.5);
}

// The gain follows the wave itself slightly, which distorts bass but leaves higher notes clean.
void testCompressedDistortion()
{
    struct Reference { double frequency, thirdPercent; };
    CompressorSettings s;
    s.peakReduction = 0.564f;
    for (const auto& r : { Reference { 50.0, 1.73 }, Reference { 100.0, 0.90 }, Reference { 1000.0, 0.11 } })
    {
        const auto h = harmonics (*make (s), r.frequency, -12.0f, 2.0);
        expectNear ("compressing at " + whole (r.frequency) + " Hz, 3rd harmonic %", 100.0 * h[3] / h[1], r.thirdPercent, 0.3);
    }
}

void testDirt()
{
    constexpr float level = -10.0f;
    auto s = settingsForReduction (8.0f, level);
    s.gainDb = 8.0f;
    const auto clean = harmonics (*make (s), kTone, level);

    auto previous = distortionPercent (clean);
    for (const auto dirt : { 1.0f, 2.0f, 3.0f, 4.0f, 5.0f })
    {
        s.dirt = dirt;
        const auto dirty = harmonics (*make (s), kTone, level);
        expectBetween ("dirt " + whole (dirt) + " distorts more than the step below, ratio", distortionPercent (dirty) / previous,
                       1.1, dirt == 1.0f ? 15.0 : 5.0);  // The first step starts from an almost clean sound.
        expectBetween ("dirt " + whole (dirt) + " roughly keeps the level, change in dB", toDb (dirty[1] / clean[1]), -4.0, 0.5);
        previous = distortionPercent (dirty);
    }

    // Jump to full at the crest of a loud low note, where the output is otherwise nearly still.
    s = {};
    auto c = make (s);
    constexpr int cycle = 960;
    constexpr int switchAt = 100 * cycle + cycle / 4;
    auto last = 0.0f, largestStep = 0.0f, stepAtSwitch = 0.0f;
    for (int i = 0; i < 102 * cycle; ++i)
    {
        if (i == switchAt)
        {
            s.dirt = 5.0f;
            c->setSettings (s);
        }
        const auto out = feed (*c, sine (kSampleRate / cycle, -6.0f, i));
        const auto step = std::abs (out - last);
        if (i >= switchAt && i < switchAt + 5)
            stepAtSwitch = std::max (stepAtSwitch, step);
        else if (i > 50 * cycle && i < switchAt)
            largestStep = std::max (largestStep, step);
        last = out;
    }
    expectBetween ("jumping to full dirt does not click: step / normal step", stepAtSwitch / largestStep, 0.0, 0.5);
}

void testStereoLink()
{
    constexpr float loudDb = -10.0f, differenceDb = 20.0f;
    const auto s = settingsForReduction (10.0f, loudDb);
    for (const auto loudLeft : { true, false })
    {
        const auto c = make (s);
        auto leftPower = 0.0, rightPower = 0.0;
        const auto total = static_cast<int> (2.0 * kSampleRate);
        for (int i = 0; i < total; ++i)
        {
            auto left = sine (kTone, loudLeft ? loudDb : loudDb - differenceDb, i);
            auto right = sine (kTone, loudLeft ? loudDb - differenceDb : loudDb, i);
            float* channels[] { &left, &right };
            c->process (channels, 2, 1);
            leftPower += i >= total / 2 ? left * left : 0.0f;
            rightPower += i >= total / 2 ? right * right : 0.0f;
        }
        const auto name = "loud " + std::string (loudLeft ? "left" : "right");
        expectNear (name + " sets the gain of both sides, reduction dB", c->getGainReductionDb(), 10.0, 0.2);
        expectNear (name + " leaves the balance alone, dB", 10.0 * std::log10 (leftPower / rightPower),
                    loudLeft ? differenceDb : -differenceDb, 0.1);
    }
}

void testRecoversFromBadSamples()
{
    for (const auto bad : { std::numeric_limits<float>::quiet_NaN(), std::numeric_limits<float>::infinity() })
    {
        auto c = make ({});
        for (int i = 0; i < 10; ++i)
            feed (*c, bad);
        expectNear ("recovers after a NaN or infinite sample, dB", toDb (harmonics (*c, kTone, -40.0f, 0.5)[1]), -40.0, 0.05);
    }
}
}

int main()
{
    testStaticCurves();
    testGain();
    testTiming();
    testBassAndTrebleAddUp();
    testUncompressedDistortion();
    testCeiling();
    testCompressedDistortion();
    testDirt();
    testStereoLink();
    testRecoversFromBadSamples();

    std::printf ("\n%d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
