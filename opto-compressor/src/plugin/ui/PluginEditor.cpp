#include "PluginEditor.h"

#include "Drawing.h"
#include "Palette.h"

namespace
{
constexpr int kWidth = 1000;
constexpr int kHeight = 300;
constexpr float kMinScale = 0.7f;
constexpr float kMaxScale = 2.0f;

constexpr float kLargeDial = 116.0f;
constexpr float kSmallDial = 46.0f;

const juce::Rectangle<int> kModeArea { 46, 92, 104, 118 };
const juce::Rectangle<int> kGainArea { 146, 60, 190, 196 };
const juce::Rectangle<int> kMeterArea { 356, 44, 288, 172 };
const juce::Rectangle<int> kPeakReductionArea { 664, 60, 190, 196 };
const juce::Rectangle<int> kDirtArea { 846, 104, 112, 100 };
const juce::Rectangle<int> kNameArea { 356, 228, 288, 22 };
const juce::Rectangle<int> kMakerArea { 356, 250, 288, 14 };
const juce::Rectangle<int> kVersionArea { 896, 279, 80, 14 };  // Clear of the resize handle.

constexpr int kPeakReductionLabels = 11;
constexpr int kGainLabels = 7;
constexpr int kDirtLabels = 6;

constexpr int kBrushSeed = 1;  // The same grain every time.
constexpr float kBrushStrength = 0.045f;
constexpr int kBrushPasses = 3;  // Finer strokes over longer ones.

constexpr float kEdge = 1.5f;      // Width of the panel's bevelled edge.

// Evenly spaced whole numbers across the parameter's range.
juce::StringArray valueScale (juce::AudioProcessorValueTreeState& state, const char* id, int count)
{
    const auto range = state.getParameterRange (id);
    juce::StringArray labels;
    for (int i = 0; i < count; ++i)
        labels.add (juce::String (juce::roundToInt (range.convertFrom0to1 (static_cast<float> (i) / static_cast<float> (count - 1)))));
    return labels;
}

void drawScrew (juce::Graphics& g, juce::Point<float> centre, float slotAngle)
{
    constexpr float radius = 8.5f;
    const auto disc = [centre] (float r) { return juce::Rectangle<float> (2.0f * r, 2.0f * r).withCentre (centre); };

    // Sunk into the panel: the rim of the hole is dark above and lit below.
    g.setGradientFill ({ juce::Colours::black.withAlpha (0.6f), centre.x, centre.y - radius - 2.0f,
                         juce::Colours::white.withAlpha (0.8f), centre.x, centre.y + radius + 2.0f, false });
    g.fillEllipse (disc (radius + 1.6f));
    g.setColour (palette::black);
    g.fillEllipse (disc (radius + 0.5f));
    drawing::spunDisc (g, centre, radius, juce::Colour::greyLevel (0.42f), juce::Colour::greyLevel (0.82f));

    for (const auto a : { slotAngle, slotAngle + juce::MathConstants<float>::halfPi })
    {
        const juce::Line<float> slot { centre.getPointOnCircumference (5.0f, a), centre.getPointOnCircumference (-5.0f, a) };
        auto litEdge = slot;
        litEdge.applyTransform (juce::AffineTransform::translation (0.0f, 0.8f));
        g.setColour (juce::Colours::white.withAlpha (0.45f));
        g.drawLine (litEdge, 2.2f);
        g.setColour (juce::Colour::greyLevel (0.08f));
        g.drawLine (slot, 2.0f);
    }
}

// Horizontal grain, drawn once at twice the size so it stays fine when the window is enlarged.
juce::Image makeBrushedMetal (int width, int height)
{
    juce::Image image (juce::Image::RGB, width, height, false);
    juce::Graphics g (image);
    g.setGradientFill ({ palette::panelLight, 0.0f, 0.0f, palette::panelDark, 0.0f, static_cast<float> (height), false });
    g.fillAll();

    juce::Random random (kBrushSeed);
    for (int pass = 1; pass <= kBrushPasses; ++pass)
        for (int y = 0; y < height; ++y)
            for (int x = -random.nextInt (width / pass); x < width;)
            {
                const auto length = (width / 12 + random.nextInt (width / 3)) / (pass * pass);
                const auto shade = random.nextBool() ? juce::Colours::white : juce::Colours::black;
                g.setColour (shade.withAlpha (random.nextFloat() * kBrushStrength));
                g.fillRect (x, y, length, 1);
                x += length;
            }

    // A broad sheen across the middle, falling away to the sides.
    juce::ColourGradient sheen { juce::Colours::black.withAlpha (0.12f), 0.0f, 0.0f,
                                 juce::Colours::black.withAlpha (0.12f), static_cast<float> (width), 0.0f, false };
    sheen.addColour (0.35, juce::Colours::white.withAlpha (0.10f));
    sheen.addColour (0.65, juce::Colours::white.withAlpha (0.10f));
    g.setGradientFill (sheen);
    g.fillAll();
    return image;
}
}

PluginEditor::Faceplate::Faceplate (juce::AudioProcessorValueTreeState& state, const IGainReductionSource& gainReduction)
    : metal (makeBrushedMetal (2 * kWidth, 2 * kHeight)),
      gain (state, ParameterIds::gain, valueScale (state, ParameterIds::gain, kGainLabels), kLargeDial),
      peakReduction (state, ParameterIds::peakReduction, valueScale (state, ParameterIds::peakReduction, kPeakReductionLabels), kLargeDial),
      dirt (state, ParameterIds::dirt, valueScale (state, ParameterIds::dirt, kDirtLabels), kSmallDial),
      mode (*dynamic_cast<juce::AudioParameterChoice*> (state.getParameter (ParameterIds::mode))),
      meter (gainReduction)
{
    setSize (kWidth, kHeight);

    const std::pair<juce::Component&, juce::Rectangle<int>> layout[] {
        { mode, kModeArea }, { gain, kGainArea }, { meter, kMeterArea }, { peakReduction, kPeakReductionArea }, { dirt, kDirtArea }
    };

    for (const auto& [component, area] : layout)
    {
        addAndMakeVisible (component);
        component.setBounds (area);
    }
}

void PluginEditor::Faceplate::paint (juce::Graphics& g)
{
    const auto area = getLocalBounds().toFloat();
    g.drawImage (metal, area);
    g.setColour (juce::Colours::white.withAlpha (0.65f));
    g.fillRect (area.withHeight (kEdge));
    g.setColour (juce::Colours::black.withAlpha (0.35f));
    g.fillRect (area.withTop (area.getBottom() - kEdge));

    juce::DropShadow (juce::Colours::black.withAlpha (0.55f), 12, { 0, 4 }).drawForRectangle (g, kMeterArea);
    g.setColour (juce::Colours::white.withAlpha (0.5f));
    g.drawRoundedRectangle (kMeterArea.toFloat().expanded (0.6f).translated (0.0f, 0.8f), 5.5f, 1.0f);

    const auto margin = 24.0f;
    drawScrew (g, { margin, 44.0f }, 0.4f);
    drawScrew (g, { margin, area.getBottom() - 44.0f }, 1.1f);
    drawScrew (g, { area.getRight() - margin, 44.0f }, 0.9f);
    drawScrew (g, { area.getRight() - margin, area.getBottom() - 44.0f }, 0.2f);

    g.setFont (palette::font (18.0f).withExtraKerningFactor (0.12f));
    drawing::printedText (g, juce::String (JucePlugin_Name).toUpperCase(), kNameArea.toFloat(), juce::Justification::centred);
    g.setFont (palette::font (10.5f).withExtraKerningFactor (0.2f));
    drawing::printedText (g, juce::String (JucePlugin_Manufacturer).toUpperCase(), kMakerArea.toFloat(), juce::Justification::centred);
    g.setFont (palette::font (10.5f));
    drawing::printedText (g, "v" JucePlugin_VersionString, kVersionArea.toFloat(), juce::Justification::centredRight);
}

PluginEditor::PluginEditor (juce::AudioProcessor& processorToEdit, Parameters& parameters, const IGainReductionSource& gainReduction)
    : AudioProcessorEditor (processorToEdit), faceplate (parameters.state, gainReduction)
{
    addAndMakeVisible (faceplate);

    setResizable (true, true);
    getConstrainer()->setFixedAspectRatio (static_cast<double> (kWidth) / kHeight);
    setResizeLimits (juce::roundToInt (kWidth * kMinScale), juce::roundToInt (kHeight * kMinScale),
                     juce::roundToInt (kWidth * kMaxScale), juce::roundToInt (kHeight * kMaxScale));
    setSize (kWidth, kHeight);
}

void PluginEditor::resized()
{
    faceplate.setTransform (juce::AffineTransform::scale (static_cast<float> (getWidth()) / kWidth));
}
