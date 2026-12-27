#include "PluginProcessor.h"
#include "core/FuzzPedal.h"
#include "ui/RenderedPanelArt.h"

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

void process (juce::AudioProcessor& plugin, juce::AudioBuffer<float>& audio)
{
    juce::MidiBuffer midi;
    for (int start = 0; start < audio.getNumSamples(); start += kBlock)
    {
        juce::AudioBuffer<float> block (audio.getArrayOfWritePointers(), audio.getNumChannels(), start,
                                        juce::jmin (kBlock, audio.getNumSamples() - start));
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

void testBypass()
{
    for (const auto rate : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        auto plugin = makePlugin (rate);
        const auto original = sine (1000.0, rate, 0.5f, static_cast<int> (rate));
        auto audio = original;
        set (*plugin, ParameterIds::bypass, 1.0f);
        process (*plugin, audio);

        const auto latency = plugin->getLatencySamples();
        auto error = 0.0f;
        for (int i = static_cast<int> (rate) / 2; i < audio.getNumSamples(); ++i)
            error = juce::jmax (error, std::abs (audio.getSample (0, i) - original.getSample (0, i - latency)));
        expectBetween ("bypassed sound is untouched, only " + juce::String (latency) + " samples late, at " + juce::String (rate) + " Hz",
                       error, 0.0, 1.0e-6);
    }

    auto plugin = makePlugin (48000.0);
    expectBetween ("the host can find the bypass", plugin->getBypassParameter() != nullptr, 1, 1);
}

// What the plugin adds that a real pedal would not: harmonics folded back into the audible range.
void testAliasing (double note, float tone, float tube, double limitDb)
{
    constexpr double rate = 44100.0;
    auto plugin = makePlugin (rate);
    set (*plugin, ParameterIds::sustain, 1.0f);
    set (*plugin, ParameterIds::tone, tone);
    set (*plugin, ParameterIds::tube, tube);
    auto audio = sine (note, rate, 0.5f, 2 * 44100);
    process (*plugin, audio);

    // For these notes every folded harmonic lands on a multiple of 100 Hz.
    auto wanted = 0.0, folded = 0.0;
    for (auto frequency = 100.0; frequency <= 20000.0; frequency += 100.0)
        (std::fmod (frequency, note) == 0.0 ? wanted : folded) += std::pow (10.0, levelDb (audio, frequency, rate) / 10.0);
    expectBetween ("audible aliasing dB, sustain 10, tone " + juce::String (tone * 10.0f) + ", tube " + juce::String (tube * 10.0f)
                       + ", " + juce::String (note) + " Hz",
                   10.0 * std::log10 (folded / wanted), -200.0, limitDb);
}

void testDefaultLevel()
{
    auto plugin = makePlugin (48000.0);
    auto audio = sine (200.0, 48000.0, 0.15f, 96000);
    const auto before = audio.getRMSLevel (0, 48000, 48000);
    process (*plugin, audio);
    expectBetween ("as it opens, loudness change in dB", juce::Decibels::gainToDecibels (audio.getRMSLevel (0, 48000, 48000) / before), -6.0, 6.0);
}

void testActivityAndState()
{
    auto plugin = makePlugin (48000.0);
    const auto& source = dynamic_cast<ITubeActivitySource&> (*plugin);
    set (*plugin, ParameterIds::sustain, 0.9f);
    set (*plugin, ParameterIds::tube, 1.0f);
    auto audio = sine (200.0, 48000.0, 0.3f, 48000);
    process (*plugin, audio);
    expectBetween ("tube glows when driven", source.getTubeActivity(), 0.5, 1.0);
    audio.clear();
    process (*plugin, audio);
    process (*plugin, audio);
    expectBetween ("tube rests in silence", source.getTubeActivity(), 0.0, 0.01);

    juce::MemoryBlock saved;
    plugin->getStateInformation (saved);
    auto restored = makePlugin (48000.0);
    restored->setStateInformation (saved.getData(), static_cast<int> (saved.getSize()));
    auto difference = 0.0f;
    for (int i = 0; i < plugin->getParameters().size(); ++i)
        difference += std::abs (plugin->getParameters()[i]->getValue() - restored->getParameters()[i]->getValue());
    expectBetween ("saved settings are restored, difference", difference, 0.0, 1.0e-5);
}

const std::pair<const char*, const char*> kDials[] { { "Sustain", ParameterIds::sustain }, { "Tone", ParameterIds::tone }, { "Mids", ParameterIds::mids },
                                                     { "Tube", ParameterIds::tube }, { "Volume", ParameterIds::volume } };

float valueOf (juce::AudioProcessor& plugin, const juce::String& id)
{
    for (auto* p : plugin.getParameters())
        if (auto* withId = dynamic_cast<juce::AudioProcessorParameterWithID*> (p); withId != nullptr && withId->paramID == id)
            return withId->getValue();
    return -1.0f;
}

void testControls()
{
    for (const auto& [title, id] : kDials)
    {
        auto plugin = makePlugin (48000.0);
        std::unique_ptr<juce::AudioProcessorEditor> editor (plugin->createEditorAndMakeActive());
        auto* dial = findSlider (*editor, title);
        expectBetween (juce::String (title) + " dial exists", dial != nullptr, 1, 1);
        if (dial == nullptr)
            continue;

        dial->setValue (7.0, juce::sendNotificationSync);
        expectBetween ("  turning it sets the parameter", valueOf (*plugin, id), 0.699, 0.701);

        pressMouse (*dial, true);
        auto* popup = findPopup (*editor);
        expectBetween ("  its value pop-up is fully visible",
                       popup != nullptr && ! popup->getBounds().isEmpty()
                           && editor->getLocalBounds().contains (editor->getLocalArea (popup, popup->getLocalBounds())), 1, 1);
        pressMouse (*dial, false);
    }

    auto plugin = makePlugin (48000.0);
    std::unique_ptr<juce::AudioProcessorEditor> editor (plugin->createEditorAndMakeActive());
    auto* footswitch = findButton (*editor, "Bypass");
    expectBetween ("footswitch exists", footswitch != nullptr, 1, 1);
    for (const auto expected : { 1.0, 0.0 })
    {
        if (footswitch == nullptr)
            return;
        footswitch->triggerClick();
        CFRunLoopRunInMode (kCFRunLoopDefaultMode, 0.2, false);
        expectBetween ("  pressing it switches the bypass", valueOf (*plugin, ParameterIds::bypass), expected, expected);
    }
}

void testPictures()
{
    const RenderedPanelArt art;
    const auto panel = art.getArea (PanelParts::background);
    expectBetween ("panel width", panel.getWidth(), 500, 500);
    expectBetween ("lamp and switch pictures", art.getFrameCount (PanelParts::footswitch), 4, 4);

    for (const juce::String part : { PanelParts::background, PanelParts::glow, PanelParts::footswitch, ParameterIds::sustain,
                                     ParameterIds::tone, ParameterIds::mids, ParameterIds::tube, ParameterIds::volume })
    {
        const auto area = art.getArea (part);
        auto bad = panel.contains (area) && ! area.isEmpty() ? 0 : 1;
        for (int i = 0; i < art.getFrameCount (part); ++i)
        {
            const auto picture = art.loadFrame (part, i);
            bad += picture.getWidth() * area.getHeight() == picture.getHeight() * area.getWidth() && picture.getWidth() >= area.getWidth() ? 0 : 1;
        }
        expectBetween (part + " has all its pictures, wrong ones", art.getFrameCount (part) > 0 ? bad : -1, 0, 0);
    }
}

// Mean difference between two pictures, from 0 to 1, inside one component.
double change (juce::Component& editor, juce::Component& part, const std::function<void()>& action)
{
    const auto area = editor.getLocalArea (&part, part.getLocalBounds());
    const auto before = editor.createComponentSnapshot (area);
    action();
    const auto after = editor.createComponentSnapshot (area);
    auto sum = 0.0;
    for (int y = 0; y < before.getHeight(); ++y)
        for (int x = 0; x < before.getWidth(); ++x)
            sum += std::abs (before.getPixelAt (x, y).getPerceivedBrightness() - after.getPixelAt (x, y).getPerceivedBrightness());
    return sum / (before.getWidth() * before.getHeight());
}

void testPictureFollowsControls()
{
    auto plugin = makePlugin (48000.0);
    std::unique_ptr<juce::AudioProcessorEditor> editor (plugin->createEditorAndMakeActive());
    for (const auto& [title, id] : kDials)
        if (auto* dial = findSlider (*editor, title))
        {
            dial->setValue (0.0, juce::sendNotificationSync);
            expectBetween (juce::String (title) + " knob turns on screen", change (*editor, *dial, [d = dial] { d->setValue (10.0, juce::sendNotificationSync); }), 0.01, 1.0);
        }
    if (auto* footswitch = findButton (*editor, "Bypass"))
        expectBetween ("lamp goes out on bypass", change (*editor, *footswitch, [footswitch] { footswitch->setToggleState (true, juce::sendNotificationSync); }), 0.002, 1.0);
}

void testDrawingSpeed()
{
    auto plugin = makePlugin (48000.0);
    const auto start = juce::Time::getMillisecondCounterHiRes();
    std::unique_ptr<juce::AudioProcessorEditor> editor (plugin->createEditorAndMakeActive());
    expectBetween ("opening the window, ms", juce::Time::getMillisecondCounterHiRes() - start, 0.0, 500.0);

    const RenderedPanelArt art;
    const auto tube = art.getArea (PanelParts::glow);
    constexpr int repeats = 30;
    const auto drawing = juce::Time::getMillisecondCounterHiRes();
    for (int i = 0; i < repeats; ++i)
        editor->createComponentSnapshot (tube, true, 2.0f);
    expectBetween ("redrawing the tube, ms", (juce::Time::getMillisecondCounterHiRes() - drawing) / repeats, 0.0, 15.0);
}

void testSpeed()
{
    auto plugin = makePlugin (48000.0);
    set (*plugin, ParameterIds::sustain, 1.0f);
    set (*plugin, ParameterIds::tube, 1.0f);
    auto audio = sine (200.0, 48000.0, 0.5f, 5 * 48000);
    const auto start = juce::Time::getMillisecondCounterHiRes();
    process (*plugin, audio);
    expectBetween ("CPU % of one core, stereo at 48 kHz", (juce::Time::getMillisecondCounterHiRes() - start) / 50.0, 0.0, 25.0);
}

void saveInterface (const juce::String& path, float tube, double windowScale)
{
    auto plugin = makePlugin (48000.0);
    set (*plugin, ParameterIds::tube, tube);
    std::unique_ptr<juce::AudioProcessorEditor> editor (plugin->createEditorAndMakeActive());
    editor->setSize (juce::roundToInt (editor->getWidth() * windowScale), juce::roundToInt (editor->getHeight() * windowScale));
    auto audio = sine (200.0, 48000.0, 0.35f, 48000);
    process (*plugin, audio);
    CFRunLoopRunInMode (kCFRunLoopDefaultMode, 1.0, false);  // Lets the tube warm up.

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
                       argc > 2 ? juce::String (argv[2]).getFloatValue() : 0.0f,
                       argc > 3 ? juce::String (argv[3]).getDoubleValue() : 1.0);
        return 0;
    }

    testBypass();
    for (const auto tone : { 0.0f, 0.5f, 1.0f })
        for (const auto note : { 1000.0, 5000.0 })
        {
            testAliasing (note, tone, 0.0f, -80.0);
            testAliasing (note, tone, 0.3f, -65.0);
            testAliasing (note, tone, 1.0f, -50.0);  // The tube clips hard here, and buries it in harmonics.
        }
    testDefaultLevel();
    testActivityAndState();
    testControls();
    testPictures();
    testPictureFollowsControls();
    testDrawingSpeed();
    testSpeed();

    std::printf ("\n%d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
