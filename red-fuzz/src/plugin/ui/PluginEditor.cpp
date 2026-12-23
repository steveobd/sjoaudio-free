#include "PluginEditor.h"

#include "Palette.h"

namespace
{
constexpr int kWidth = 500;
constexpr int kHeight = 600;
constexpr float kMinScale = 0.7f;
constexpr float kMaxScale = 2.0f;
constexpr float kCorner = 16.0f;

const juce::Rectangle<int> kEnclosure { 24, 176, 452, 404 };
const juce::Rectangle<int> kTubeArea { 150, 6, 200, 176 };
const juce::Rectangle<int> kSustainArea { 36, 200, 107, 124 };
const juce::Rectangle<int> kToneArea { 143, 200, 107, 124 };
const juce::Rectangle<int> kTubeKnobArea { 250, 200, 107, 124 };
const juce::Rectangle<int> kVolumeArea { 357, 200, 107, 124 };
const juce::Rectangle<int> kNameArea { 24, 344, 452, 62 };
const juce::Rectangle<int> kMakerArea { 24, 408, 452, 18 };
const juce::Rectangle<int> kFootswitchArea { 200, 446, 100, 114 };
const juce::Rectangle<int> kVersionArea { 372, 556, 88, 14 };
}

PluginEditor::Pedal::Pedal (juce::AudioProcessorValueTreeState& state, const ITubeActivitySource& tubeActivity)
    : tubeOnTop (tubeActivity),
      sustain (state, ParameterIds::sustain),
      tone (state, ParameterIds::tone),
      tube (state, ParameterIds::tube),
      volume (state, ParameterIds::volume),
      footswitch (state)
{
    setSize (kWidth, kHeight);

    const std::pair<juce::Component&, juce::Rectangle<int>> layout[] {
        { tubeOnTop, kTubeArea }, { sustain, kSustainArea }, { tone, kToneArea },
        { tube, kTubeKnobArea }, { volume, kVolumeArea }, { footswitch, kFootswitchArea }
    };

    for (const auto& [component, area] : layout)
    {
        addAndMakeVisible (component);
        component.setBounds (area);
    }
}

void PluginEditor::Pedal::paint (juce::Graphics& g)
{
    const auto area = getLocalBounds().toFloat();
    g.setGradientFill ({ palette::benchTop, 0.0f, 0.0f, palette::benchBottom, 0.0f, area.getBottom(), false });
    g.fillRect (area);

    const auto box = kEnclosure.toFloat();
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.fillRoundedRectangle (box.translated (0.0f, 7.0f), kCorner);
    g.setGradientFill ({ palette::enclosureTop, 0.0f, box.getY(), palette::enclosureBottom, 0.0f, box.getBottom(), false });
    g.fillRoundedRectangle (box, kCorner);
    g.setColour (juce::Colours::white.withAlpha (0.16f));
    g.drawRoundedRectangle (box.reduced (1.0f), kCorner, 1.5f);
    g.setColour (palette::print.withAlpha (0.8f));
    g.drawRoundedRectangle (box.reduced (9.0f), kCorner - 6.0f, 1.5f);

    g.setColour (palette::print);
    g.setFont (palette::font (56.0f).withExtraKerningFactor (0.04f));
    g.drawText (juce::String (JucePlugin_Name).toUpperCase(), kNameArea, juce::Justification::centred, false);
    g.setFont (palette::font (12.0f).withExtraKerningFactor (0.25f));
    g.drawText (juce::String (JucePlugin_Manufacturer).toUpperCase(), kMakerArea, juce::Justification::centred, false);
    g.setColour (palette::print.withAlpha (0.7f));
    g.setFont (palette::font (10.5f));
    g.drawText ("v" JucePlugin_VersionString, kVersionArea, juce::Justification::centredRight, false);
}

PluginEditor::PluginEditor (juce::AudioProcessor& processorToEdit, Parameters& parameters, const ITubeActivitySource& tubeActivity)
    : AudioProcessorEditor (processorToEdit), pedal (parameters.state, tubeActivity)
{
    addAndMakeVisible (pedal);

    setResizable (true, true);
    getConstrainer()->setFixedAspectRatio (static_cast<double> (kWidth) / kHeight);
    setResizeLimits (juce::roundToInt (kWidth * kMinScale), juce::roundToInt (kHeight * kMinScale),
                     juce::roundToInt (kWidth * kMaxScale), juce::roundToInt (kHeight * kMaxScale));
    setSize (kWidth, kHeight);
}

void PluginEditor::resized()
{
    pedal.setTransform (juce::AffineTransform::scale (static_cast<float> (getWidth()) / kWidth));
}
