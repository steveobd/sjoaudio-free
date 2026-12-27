#include "PluginEditor.h"

namespace
{
constexpr float kMinScale = 0.7f;
constexpr float kMaxScale = 2.0f;

// The version is written on the front side of the box, so that a new version needs no new pictures.
const juce::Rectangle<int> kVersionArea { 362, 552, 100, 12 };
const juce::Colour kVersionColour { 0xb3f1e3c2 };
constexpr float kVersionHeight = 10.5f;
}

PluginEditor::Pedal::Pedal (juce::AudioProcessorValueTreeState& state, const ITubeActivitySource& tubeActivity)
    : background (art.loadFrame (PanelParts::background, 0)),
      tubeOnTop (tubeActivity, art),
      sustain (state, ParameterIds::sustain, art),
      tone (state, ParameterIds::tone, art),
      mids (state, ParameterIds::mids, art),
      tube (state, ParameterIds::tube, art),
      volume (state, ParameterIds::volume, art),
      footswitch (state, art)
{
    setBounds (art.getArea (PanelParts::background));
    for (auto* part : std::initializer_list<juce::Component*> { &tubeOnTop, &sustain, &tone, &mids, &tube, &volume, &footswitch })
        addAndMakeVisible (part);
}

void PluginEditor::Pedal::paint (juce::Graphics& g)
{
    drawFrame (g, *this, background);

    g.setColour (kVersionColour);
    g.setFont (juce::Font (juce::FontOptions (kVersionHeight, juce::Font::bold)));
    g.drawText ("v" JucePlugin_VersionString, kVersionArea, juce::Justification::centredRight, false);
}

PluginEditor::PluginEditor (juce::AudioProcessor& processorToEdit, Parameters& parameters, const ITubeActivitySource& tubeActivity)
    : AudioProcessorEditor (processorToEdit), pedal (parameters.state, tubeActivity)
{
    addAndMakeVisible (pedal);

    const auto width = static_cast<float> (pedal.getWidth()), height = static_cast<float> (pedal.getHeight());
    setResizable (true, true);
    getConstrainer()->setFixedAspectRatio (width / height);
    setResizeLimits (juce::roundToInt (width * kMinScale), juce::roundToInt (height * kMinScale),
                     juce::roundToInt (width * kMaxScale), juce::roundToInt (height * kMaxScale));
    setSize (pedal.getWidth(), pedal.getHeight());
}

void PluginEditor::resized()
{
    pedal.setTransform (juce::AffineTransform::scale (static_cast<float> (getWidth()) / static_cast<float> (pedal.getWidth())));
}
