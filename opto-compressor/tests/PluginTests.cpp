#include "PluginProcessor.h"
#include "core/OptoCell.h"
#include "core/OptoCompressor.h"
#include "core/TubeAmplifier.h"

#include <juce_audio_processors/juce_audio_processors.h>

#include <CoreFoundation/CoreFoundation.h>
#include <cstdio>

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter();

namespace
{
constexpr int kBlock = 512;
int failures = 0;

void expectBetween (const juce::String& what, double actual, double low, double high)
{
    const bool ok = actual >= low && actual <= high;
    std::printf ("%s  %s: %g (expected %g to %g)\n", ok ? "ok  " : "FAIL", what.toRawUTF8(), actual, low, high);
    failures += ok ? 0 : 1;
}

std::unique_ptr<juce::AudioProcessor> makePlugin (double sampleRate)
{
    std::unique_ptr<juce::AudioProcessor> plugin (createPluginFilter());
    plugin->setRateAndBufferSizeDetails (sampleRate, kBlock);
    plugin->prepareToPlay (sampleRate, kBlock);
    return plugin;
}

void set (juce::AudioProcessor& plugin, const juce::String& id, float normalised)
{
    for (auto* p : plugin.getParameters())
        if (auto* withId = dynamic_cast<juce::AudioProcessorParameterWithID*> (p); withId != nullptr && withId->paramID == id)
            return withId->setValueNotifyingHost (normalised);

    expectBetween ("parameter exists: " + id, 0, 1, 1);
}

void process (juce::AudioProcessor& plugin, juce::AudioBuffer<float>& audio, bool bypassed)
{
    juce::MidiBuffer midi;
    for (int start = 0; start < audio.getNumSamples(); start += kBlock)
    {
        juce::AudioBuffer<float> block (audio.getArrayOfWritePointers(), audio.getNumChannels(), start,
                                        juce::jmin (kBlock, audio.getNumSamples() - start));
        if (bypassed)
            plugin.processBlockBypassed (block, midi);
        else
            plugin.processBlock (block, midi);
    }
}

juce::AudioBuffer<float> sine (double frequency, double sampleRate, float level, int length)
{
    juce::AudioBuffer<float> audio (2, length);
    for (int i = 0; i < length; ++i)
        for (int ch = 0; ch < 2; ++ch)
            audio.setSample (ch, i, level * static_cast<float> (std::sin (juce::MathConstants<double>::twoPi * frequency * i / sampleRate)));
    return audio;
}

// Level of one frequency over the last second. Use whole-number frequencies.
double levelDb (const juce::AudioBuffer<float>& audio, double frequency, double sampleRate)
{
    const auto count = static_cast<int> (sampleRate);
    const auto first = audio.getNumSamples() - count;
    auto re = 0.0, im = 0.0;
    for (int i = 0; i < count; ++i)
    {
        const auto phase = juce::MathConstants<double>::twoPi * frequency * i / sampleRate;
        re += audio.getSample (0, first + i) * std::cos (phase);
        im += audio.getSample (0, first + i) * std::sin (phase);
    }
    return 20.0 * std::log10 (2.0 * std::hypot (re, im) / count + 1.0e-12);
}

void testLatencyAndBypass()
{
    for (const auto rate : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        const auto name = " at " + juce::String (rate / 1000.0) + " kHz";
        const auto quiet = sine (1000.0, rate, 0.003f, static_cast<int> (rate));

        for (const auto bypassed : { false, true })
        {
            auto plugin = makePlugin (rate);
            auto audio = quiet;
            process (*plugin, audio, bypassed);

            const auto latency = plugin->getLatencySamples();
            auto error = 0.0f;
            for (int i = static_cast<int> (rate) / 2; i < audio.getNumSamples(); ++i)
                error = juce::jmax (error, std::abs (audio.getSample (0, i) - quiet.getSample (0, i - latency)));

            expectBetween (juce::String (bypassed ? "bypass" : "quiet audio") + " lines up with the reported latency of "
                               + juce::String (latency) + name + ", error dB",
                           20.0 * std::log10 (error / 0.003 + 1.0e-9), -200.0, bypassed ? -120.0 : -40.0);
        }
    }
}

void testFrequencyResponse()
{
    auto plugin = makePlugin (44100.0);
    for (const auto frequency : { 30.0, 1000.0, 18000.0 })
    {
        auto audio = sine (frequency, 44100.0, 0.003f, 2 * 44100);
        process (*plugin, audio, false);
        expectBetween ("quiet response in dB at " + juce::String (frequency) + " Hz",
                       levelDb (audio, frequency, 44100.0) - 20.0 * std::log10 (0.003), -0.5, 0.5);
    }
}

void testAliasing (float dirt, float peakReduction)
{
    // Every harmonic of 15 kHz is out of range at 44.1 kHz, so anything but 15 kHz in the output is aliasing.
    constexpr double rate = 44100.0;
    constexpr int length = 6 * 44100;  // The gain must settle first: its slow drift would count as aliasing.
    const auto worst = [] (const juce::AudioBuffer<float>& audio)
    {
        const auto count = static_cast<int> (rate);
        const auto toneDb = levelDb (audio, 15000.0, rate);
        auto power = 0.0;  // In double: the float in getRMSLevel hides anything below about -70 dB.
        for (int i = audio.getNumSamples() - count; i < audio.getNumSamples(); ++i)
            power += juce::square (static_cast<double> (audio.getSample (0, i))) / count;
        const auto tonePower = std::pow (10.0, toneDb / 10.0) / 2.0;
        return 10.0 * std::log10 (juce::jmax (1.0e-20, power - tonePower) / tonePower);
    };

    auto plugin = makePlugin (rate);
    set (*plugin, ParameterIds::dirt, dirt / 5.0f);
    set (*plugin, ParameterIds::mode, 1.0f);
    set (*plugin, ParameterIds::peakReduction, peakReduction);
    auto audio = sine (15000.0, rate, 1.0f, length);
    process (*plugin, audio, false);

    CompressorSettings s;
    s.peakReduction = peakReduction;
    s.mode = Mode::limit;
    s.dirt = dirt;
    OptoCompressor plain (std::make_unique<OptoCell>(), std::make_unique<TubeAmplifier>());
    plain.setSettings (s);
    plain.prepare (rate, kBlock, 2);
    auto plainAudio = sine (15000.0, rate, 1.0f, length);
    plain.process (plainAudio.getArrayOfWritePointers(), 2, plainAudio.getNumSamples());

    const auto name = "full-scale 15 kHz, dirt " + juce::String (dirt) + ", peak reduction " + juce::String (100.0f * peakReduction);
    expectBetween ("total aliasing dB, " + name, worst (audio), -200.0, -60.0);
    expectBetween ("  improvement from oversampling, dB", worst (plainAudio) - worst (audio), 20.0, 200.0);
}

void testMeter()
{
    for (const auto mode : { 0.0f, 1.0f })
        for (const auto peakReduction : { 0.3f, 0.6f, 1.0f })
            for (const auto inputDb : { -20.0, -12.0, -6.0, 0.0 })
            {
                auto plugin = makePlugin (48000.0);
                set (*plugin, ParameterIds::mode, mode);
                set (*plugin, ParameterIds::peakReduction, peakReduction);
                auto audio = sine (1000.0, 48000.0, juce::Decibels::decibelsToGain (static_cast<float> (inputDb)), 3 * 48000);
                process (*plugin, audio, false);
                const auto drop = inputDb - levelDb (audio, 1000.0, 48000.0);
                expectBetween ("meter minus the real drop of " + juce::String (drop, 1) + " dB, "
                                   + juce::String (mode > 0.0f ? "limit" : "compress") + ", input " + juce::String (inputDb) + " dBFS",
                               dynamic_cast<IGainReductionSource&> (*plugin).getGainReductionDb() - drop, -0.3, 0.3);
            }
}

void testState()
{
    auto plugin = makePlugin (48000.0);
    set (*plugin, ParameterIds::mode, 1.0f);
    set (*plugin, ParameterIds::peakReduction, 0.6f);

    juce::MemoryBlock saved;
    plugin->getStateInformation (saved);
    auto restored = makePlugin (48000.0);
    restored->setStateInformation (saved.getData(), static_cast<int> (saved.getSize()));
    auto difference = 0.0f;
    for (int i = 0; i < plugin->getParameters().size(); ++i)
        difference += std::abs (plugin->getParameters()[i]->getValue() - restored->getParameters()[i]->getValue());
    expectBetween ("saved settings are restored, difference", difference, 0.0, 1.0e-5);
}

juce::Button* findButton (juce::Component& parent, const juce::String& title)
{
    for (auto* child : parent.getChildren())
    {
        if (auto* button = dynamic_cast<juce::Button*> (child); button != nullptr && button->getTitle() == title)
            return button;
        if (auto* found = findButton (*child, title))
            return found;
    }
    return nullptr;
}

void testModeSwitch()
{
    auto plugin = makePlugin (48000.0);
    std::unique_ptr<juce::AudioProcessorEditor> editor (plugin->createEditorAndMakeActive());
    auto* lever = findButton (*editor, "Mode");
    expectBetween ("mode switch exists", lever != nullptr, 1, 1);
    if (lever == nullptr)
        return;

    for (const auto expected : { 1, 0 })
    {
        lever->triggerClick();
        CFRunLoopRunInMode (kCFRunLoopDefaultMode, 0.2, false);
        for (auto* p : plugin->getParameters())
            if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (p))
                expectBetween ("  clicking it changes the mode", choice->getIndex(), expected, expected);
        expectBetween ("  and moves the lever", lever->getToggleState() ? 1 : 0, expected, expected);
    }
}

double dirtValue (juce::AudioProcessor& plugin)
{
    for (auto* p : plugin.getParameters())
        if (auto* dirt = dynamic_cast<juce::AudioParameterFloat*> (p); dirt != nullptr && dirt->paramID == ParameterIds::dirt)
            return dirt->get();
    return -1.0;
}

juce::Slider* findSlider (juce::Component& parent, const juce::String& title)
{
    for (auto* child : parent.getChildren())
    {
        if (auto* slider = dynamic_cast<juce::Slider*> (child); slider != nullptr && slider->getTitle() == title)
            return slider;
        if (auto* found = findSlider (*child, title))
            return found;
    }
    return nullptr;
}

void testDirtDial()
{
    auto plugin = makePlugin (48000.0);
    std::unique_ptr<juce::AudioProcessorEditor> editor (plugin->createEditorAndMakeActive());
    auto* dial = findSlider (*editor, "Dirt");
    expectBetween ("dirt starts at zero", dirtValue (*plugin), 0, 0);
    expectBetween ("dirt dial exists", dial != nullptr, 1, 1);

    for (const auto value : { 5.0, 2.5, 0.0 })
    {
        if (dial == nullptr)
            return;
        dial->setValue (value, juce::sendNotificationSync);
        expectBetween ("  turning the dial sets dirt", dirtValue (*plugin), value - 0.001, value + 0.001);
    }
}

juce::BubbleComponent* findPopup (juce::Component& parent)
{
    for (auto* child : parent.getChildren())
    {
        if (auto* popup = dynamic_cast<juce::BubbleComponent*> (child))
            return popup;
        if (auto* found = findPopup (*child))
            return found;
    }
    return nullptr;
}

void pressMouse (juce::Component& target, bool down)
{
    const auto now = juce::Time::getCurrentTime();
    const auto centre = target.getLocalBounds().getCentre().toFloat();
    const juce::MouseEvent event (juce::Desktop::getInstance().getMainMouseSource(), centre,
                                  juce::ModifierKeys::leftButtonModifier, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
                                  &target, &target, now, centre, now, 1, false);
    down ? target.mouseDown (event) : target.mouseUp (event);
}

void testValuePopupsFit()
{
    for (const auto* title : { "Peak Reduction", "Gain", "Dirt" })
    {
        auto plugin = makePlugin (48000.0);
        std::unique_ptr<juce::AudioProcessorEditor> editor (plugin->createEditorAndMakeActive());
        auto* dial = findSlider (*editor, title);
        pressMouse (*dial, true);
        auto* popup = findPopup (*editor);
        const auto fits = popup != nullptr && ! popup->getBounds().isEmpty()
                       && popup->getParentComponent()->getLocalBounds().contains (popup->getBounds())
                       && editor->getLocalBounds().contains (editor->getLocalArea (popup, popup->getLocalBounds()));
        expectBetween (juce::String (title) + " value pop-up is fully visible", fits, 1, 1);
        pressMouse (*dial, false);
    }
}

void testSpeed()
{
    auto plugin = makePlugin (48000.0);
    auto audio = sine (1000.0, 48000.0, 0.5f, 10 * 48000);
    const auto start = juce::Time::getMillisecondCounterHiRes();
    process (*plugin, audio, false);
    expectBetween ("CPU % of one core, stereo at 48 kHz", (juce::Time::getMillisecondCounterHiRes() - start) / 100.0, 0.0, 10.0);
}

void saveInterface (const juce::String& path, float mode)
{
    auto plugin = makePlugin (48000.0);
    set (*plugin, ParameterIds::mode, mode);
    set (*plugin, ParameterIds::dirt, mode);
    set (*plugin, ParameterIds::peakReduction, 0.55f);
    std::unique_ptr<juce::AudioProcessorEditor> editor (plugin->createEditorAndMakeActive());
    auto audio = sine (1000.0, 48000.0, 0.35f, 48000);
    process (*plugin, audio, false);
    CFRunLoopRunInMode (kCFRunLoopDefaultMode, 1.0, false);  // Lets the meter needle settle.

    juce::File file (path);
    file.deleteFile();
    juce::FileOutputStream stream (file);
    juce::PNGImageFormat().writeImageToStream (editor->createComponentSnapshot (editor->getLocalBounds(), true, 2.0f), stream);
}
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI juce;

    if (argc > 1)
    {
        saveInterface (juce::File::getCurrentWorkingDirectory().getChildFile (argv[1]).getFullPathName(),
                       argc > 2 ? juce::String (argv[2]).getFloatValue() : 0.0f);
        return 0;
    }

    testLatencyAndBypass();
    testFrequencyResponse();
    for (const auto peakReduction : { 0.0f, 1.0f })  // Dirt aliases most without compression in front of it.
        for (const auto dirt : { 0.0f, 1.0f, 3.0f, 5.0f })
            testAliasing (dirt, peakReduction);
    testMeter();
    testState();
    testModeSwitch();
    testDirtDial();
    testValuePopupsFit();
    testSpeed();

    std::printf ("\n%d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
