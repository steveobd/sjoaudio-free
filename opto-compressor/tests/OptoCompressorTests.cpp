#include "core/Decibels.h"
#include "core/OptoCell.h"
#include "core/OptoCompressor.h"
#include "core/TubeAmplifier.h"

#include <array>
#include <cstdio>
#include <deque>
#include <limits>
#include <numbers>
#include <string>
#include <vector>

namespace
{
constexpr double kSampleRate = 96000.0;  // The rate the hardware's timing was measured at.
constexpr double kTone = 1000.0;
const OptoCompressorModel kModel;

// Peak level of a sine at 0 dBu. The measurements put +4 dBu at -18 dBFS.
constexpr float kZeroDbuInDbfs = -22.0f;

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

struct Unit
{
    std::unique_ptr<ICompressor> compressor;
    const IGainCell* cell;  // Owned by the compressor. Its reduction leaves out the level lost to its distortion.
};

Unit makeUnit (const CompressorSettings& s)
{
    auto cell = std::make_unique<OptoCell>();
    const auto* cellView = cell.get();
    auto c = std::make_unique<OptoCompressor> (std::move (cell), std::make_unique<TubeAmplifier>());
    c->setSettings (s);
    c->prepare (kSampleRate, 1, 2);
    return { std::move (c), cellView };
}

std::unique_ptr<ICompressor> make (const CompressorSettings& s) { return makeUnit (s).compressor; }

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

using Reading = float (*) (const Unit&);
float cellReductionDb (const Unit& unit) { return unit.cell->getGainReductionDb(); }
float levelDropDb (const Unit& unit) { return unit.compressor->getGainReductionDb(); }

float settledReductionDb (const CompressorSettings& s, float levelDb, Reading reading = cellReductionDb)
{
    const auto unit = makeUnit (s);
    feedSine (*unit.compressor, kTone, levelDb, 2.0);
    return reading (unit);
}

// Turns Peak Reduction up until the reading settles at the given gain reduction.
CompressorSettings settingsForReduction (float reductionDb, float levelDb, Reading reading = cellReductionDb)
{
    CompressorSettings low, high;
    high.peakReduction = 1.0f;
    for (int i = 0; i < 12; ++i)
    {
        auto middle = low;
        middle.peakReduction = 0.5f * (low.peakReduction + high.peakReduction);
        (settledReductionDb (middle, levelDb, reading) > reductionDb ? high : low) = middle;
    }
    return low;
}

void testStaticCurves()
{
    for (const auto mode : { Mode::compress, Mode::limit })
    {
        const auto name = std::string (mode == Mode::compress ? "compress" : "limit");
        CompressorSettings s;
        s.mode = mode;
        expectNear (name + ", Peak Reduction at 0 leaves a full-scale tone alone, dB", settledReductionDb (s, 0.0f), 0.0, 0.3);

        s.peakReduction = 1.0f;
        const auto rise = 10.0 - (settledReductionDb (s, 0.0f) - settledReductionDb (s, -10.0f));
        const auto ratio = kModel.curves[static_cast<size_t> (mode)].ratio;
        expectNear (name + " ratio", 10.0 / rise, ratio, ratio * 0.05);

        auto previous = -1.0f;
        for (const auto peakReduction : { 0.2f, 0.4f, 0.6f, 0.8f, 1.0f })
        {
            s.peakReduction = peakReduction;
            const auto reduction = settledReductionDb (s, 0.0f);
            expectBetween (name + ", turning Peak Reduction to " + whole (100.0 * peakReduction) + " compresses more, dB added",
                           reduction - previous, 0.5, 30.0);
            previous = reduction;
        }
    }
}

void testGain()
{
    CompressorSettings s;
    expectNear ("a quiet tone passes at unity gain, dB", toDb (harmonics (*make (s), kTone, -50.0f, 0.5)[1]), -50.0, 0.05);
    s.gainDb = 12.0f;
    expectNear ("gain is plain gain, dB", toDb (harmonics (*make (s), kTone, -50.0f, 0.5)[1]), -38.0, 0.05);
}

// The hardware measurement, repeated step by step. A 1 kHz tone jumps from -18 to -6 dBFS and back. A peak-hold
// envelope with a 2 ms window has settled once it changes by less than a set share of its fastest change, for 10 ms.
struct SettlingTimes { double attackMs, releaseMs; };

SettlingTimes measureSettling (const CompressorSettings& s)
{
    constexpr float quietDb = -18.0f, loudDb = -6.0f;
    constexpr double sectionSeconds = 4.0, windowSeconds = 0.002, stableSeconds = 0.01;
    constexpr double attackShare = 0.01, releaseShare = 0.001;
    constexpr int warmUpPasses = 1;

    const auto section = static_cast<size_t> (sectionSeconds * kSampleRate);
    const auto window = static_cast<size_t> (windowSeconds * kSampleRate);
    auto c = make (s);
    std::vector<float> change (3 * section);

    for (int pass = 0; pass <= warmUpPasses; ++pass)
    {
        std::deque<std::pair<size_t, float>> held;
        auto previous = 0.0f;
        for (size_t i = 0; i < change.size(); ++i)
        {
            const auto loud = i >= section && i < 2 * section;
            const auto out = feed (*c, sine (kTone, loud ? loudDb : quietDb, static_cast<int> (i)));
            while (! held.empty() && held.back().second <= out)
                held.pop_back();
            held.emplace_back (i, out);
            if (held.front().first + window <= i)
                held.pop_front();
            change[i] = std::abs (held.front().second - previous);
            previous = held.front().second;
        }
    }

    auto fastest = 0.0f;
    for (size_t i = section; i < change.size(); ++i)
        fastest = std::max (fastest, change[i]);

    const auto settledAfterMs = [&] (size_t start, double share)
    {
        size_t stable = 0;
        for (size_t i = start; i < change.size(); ++i)
        {
            stable = change[i] < share * fastest ? stable + 1 : 0;
            if (stable >= static_cast<size_t> (stableSeconds * kSampleRate))
                return 1000.0 * static_cast<double> (i + 1 - stable - start) / kSampleRate;
        }
        return std::numeric_limits<double>::infinity();
    };
    return { settledAfterMs (section, attackShare), settledAfterMs (2 * section, releaseShare) };
}

// The range spans six real units. The gain reduction they were measured at was not stated, so this covers usual depths.
void testTimingMatchesHardware()
{
    for (const auto reductionDb : { 6.0f, 9.0f, 11.0f })
    {
        const auto times = measureSettling (settingsForReduction (reductionDb, -6.0f, levelDropDb));
        const auto depth = ", " + whole (reductionDb) + " dB of real level drop, ms";
        expectBetween ("attack settling time vs hardware range" + depth, times.attackMs, 33.0, 81.0);
        expectBetween ("release settling time vs hardware range" + depth, times.releaseMs, 449.0, 1670.0);
    }
}

void testProgramDependentRelease()
{
    // Seconds for gain reduction to fall to the given share of where it started.
    const auto recover = [] (float reductionDb, double loudSeconds, float share)
    {
        const auto unit = makeUnit (settingsForReduction (reductionDb, 0.0f));
        feedSine (*unit.compressor, kTone, 0.0f, loudSeconds);
        const auto target = share * unit.cell->getGainReductionDb();
        int samples = 0;
        for (; unit.cell->getGainReductionDb() > target; ++samples)
            feed (*unit.compressor, 0.0f);
        return samples / kSampleRate;
    };

    const auto half = recover (10.0f, 4.0, 0.5f);
    const auto most = recover (10.0f, 4.0, 0.1f);
    expectBetween ("the release tail is slow: time to 90% / time to half", most / half, 5.0, 20.0);
    expectBetween ("release after 4 s is this many times slower than after 50 ms", most / recover (10.0f, 0.05, 0.1f), 1.5, 10.0);
    expectBetween ("release after 20 dB is this many times slower than after 3 dB",
                   recover (20.0f, 4.0, 0.1f) / recover (3.0f, 4.0, 0.1f), 1.1, 3.0);
}

// One real unit with no compression. Percentages at 0, +9 and +16 dBu.
void testUncompressedDistortionMatchesHardware()
{
    struct Measurement { float dbu; double hardwarePercent; };
    for (const auto& m : { Measurement { 0.0f, 0.20 }, Measurement { 9.0f, 0.50 }, Measurement { 16.0f, 0.90 } })
    {
        const auto h = harmonics (*make ({}), kTone, kZeroDbuInDbfs + m.dbu);
        const auto name = "uncompressed at +" + whole (m.dbu) + " dBu";
        expectNear (name + ", distortion %", distortionPercent (h), m.hardwarePercent, 0.15 * m.hardwarePercent);
        expectBetween (name + ", 2nd harmonic is strongest: 2nd / 3rd", h[2] / h[3], 2.0, 1000.0);
        expectNear (name + ", no DC offset", h[0], 0.0, 1.0e-4);
    }
}

// The same unit at +12 dBu with its meter showing 8 dB of gain reduction.
void testCompressedDistortionMatchesHardware()
{
    constexpr float level = kZeroDbuInDbfs + 12.0f;
    const auto s = settingsForReduction (8.0f, level);

    struct Measurement { double frequency, hardwarePercent; };
    for (const auto& m : { Measurement { 1000.0, 2.64 }, Measurement { 125.0, 2.13 } })
    {
        const auto h = harmonics (*make (s), m.frequency, level);
        const auto name = "compressing at " + whole (m.frequency) + " Hz";
        expectNear (name + ", distortion %", distortionPercent (h), m.hardwarePercent, 0.2 * m.hardwarePercent);
        expectBetween (name + ", 3rd harmonic is strongest: 3rd / 2nd", h[3] / h[2], 2.0, 1000.0);
        for (size_t odd = 5; odd < h.size(); odd += 2)
            expectBetween (name + ", long odd series: harmonic " + whole (static_cast<double> (odd)) + " vs 3rd, dB",
                           toDb (h[odd] / h[3]), -45.0, -10.0);
    }
}

// Six real units at +4 dBu and 6 dB of gain reduction. The range is from the cleanest unit to the dirtiest.
void testCompressedDistortionIsWithinUnitRange()
{
    struct Range { double frequency, low, high; };
    const auto s = settingsForReduction (6.0f, kZeroDbuInDbfs + 4.0f);
    for (const auto& r : { Range { 63.0, 0.08, 3.07 }, Range { 125.0, 0.81, 3.35 }, Range { 250.0, 0.75, 3.61 },
                           Range { 500.0, 0.84, 3.89 }, Range { 1000.0, 0.94, 4.22 } })
        expectBetween ("6 dB of reduction at " + whole (r.frequency) + " Hz, distortion % vs six units",
                       distortionPercent (harmonics (*make (s), r.frequency, kZeroDbuInDbfs + 4.0f)), r.low, r.high);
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
        expectBetween ("dirt " + whole (dirt) + " distorts more than the step below, ratio", distortionPercent (dirty) / previous, 1.1, 5.0);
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

// Both sides always share one gain. The balance still moves a little, because the cell's own distortion
// trims the louder side's peaks. That is under 1.5 dB at a normal level and under 3 dB at full scale.
void testStereoLink()
{
    constexpr float differenceDb = 20.0f;
    struct Case { float loudDb, toleranceDb; };

    for (const auto& test : { Case { -10.0f, 1.5f }, Case { 0.0f, 3.0f } })
    {
        const auto s = settingsForReduction (10.0f, test.loudDb);
        for (const auto loudLeft : { true, false })
        {
            const auto quietDb = test.loudDb - differenceDb;
            const auto unit = makeUnit (s);
            auto leftPower = 0.0, rightPower = 0.0;
            const auto total = static_cast<int> (2.0 * kSampleRate);
            for (int i = 0; i < total; ++i)
            {
                auto left = sine (kTone, loudLeft ? test.loudDb : quietDb, i);
                auto right = sine (kTone, loudLeft ? quietDb : test.loudDb, i);
                float* channels[] { &left, &right };
                unit.compressor->process (channels, 2, 1);
                leftPower += i >= total / 2 ? left * left : 0.0f;
                rightPower += i >= total / 2 ? right * right : 0.0f;
            }
            const auto name = "loud " + std::string (loudLeft ? "left" : "right") + " at " + whole (test.loudDb) + " dBFS";
            expectNear (name + " turns both sides down by the same amount, dB", unit.cell->getGainReductionDb(), 10.0, 0.2);
            expectNear (name + ", balance in dB", 10.0 * std::log10 (leftPower / rightPower),
                        loudLeft ? differenceDb : -differenceDb, test.toleranceDb);
        }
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
    testTimingMatchesHardware();
    testProgramDependentRelease();
    testUncompressedDistortionMatchesHardware();
    testCompressedDistortionMatchesHardware();
    testCompressedDistortionIsWithinUnitRange();
    testDirt();
    testStereoLink();
    testRecoversFromBadSamples();

    std::printf ("\n%d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
