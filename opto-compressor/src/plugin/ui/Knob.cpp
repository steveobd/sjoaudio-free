#include "Knob.h"

#include "Drawing.h"
#include "Palette.h"

#include <cmath>

namespace
{
constexpr auto kPi = juce::MathConstants<float>::pi;
constexpr float kStartAngle = -0.78f * kPi;
constexpr float kEndAngle = 0.78f * kPi;
constexpr int kFlutes = 28;
constexpr int kGripPoints = kFlutes * 12;
constexpr float kFluteDepth = 0.045f;
constexpr float kDialInset = 4.0f;
constexpr float kCapProportion = 0.76f;
constexpr float kCaptionHeight = 16.0f;

float angleAt (float proportion) { return juce::jmap (proportion, kStartAngle, kEndAngle); }
}

Knob::Dial::Dial() : juce::Slider (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox)
{
    setRotaryParameters ({ kStartAngle + 2.0f * kPi, kEndAngle + 2.0f * kPi, true });
}

void Knob::Dial::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat().reduced (kDialInset);
    const auto centre = bounds.getCentre();
    const auto radius = bounds.getWidth() * 0.5f;
    const auto angle = angleAt (static_cast<float> (valueToProportionOfLength (getValue())));

    // The fluted grip turns with the knob, while the light on it stays put.
    juce::Path grip;
    for (int i = 0; i < kGripPoints; ++i)
    {
        const auto a = 2.0f * kPi * static_cast<float> (i) / kGripPoints;
        const auto depth = kFluteDepth * (0.5f - 0.5f * std::cos (a * kFlutes));
        const auto point = centre.getPointOnCircumference (radius * (1.0f - depth), angle + a);
        i == 0 ? grip.startNewSubPath (point) : grip.lineTo (point);
    }
    grip.closeSubPath();
    g.setGradientFill ({ palette::gripLight, centre.x, bounds.getY(), palette::black, centre.x, bounds.getBottom(), false });
    g.fillPath (grip);

    for (int i = 0; i < kFlutes; ++i)
    {
        const auto a = angle + 2.0f * kPi * (static_cast<float> (i) + 0.5f) / kFlutes;
        const juce::Line<float> groove { centre.getPointOnCircumference (radius * kCapProportion, a),
                                         centre.getPointOnCircumference (radius * (1.0f - kFluteDepth), a) };
        g.setColour (juce::Colours::black.withAlpha (0.55f));
        g.drawLine (groove, radius * 0.05f);

        const auto ridge = a + kPi / kFlutes;
        g.setColour (juce::Colours::white.withAlpha (0.03f + 0.15f * juce::jmax (0.0f, std::cos (ridge))));
        g.drawLine ({ centre.getPointOnCircumference (radius * kCapProportion, ridge),
                      centre.getPointOnCircumference (radius * 0.97f, ridge) }, radius * 0.03f);
    }

    // The cap stands proud of the grip, with a bevel that catches the light along its top edge.
    const auto capRadius = radius * kCapProportion;
    const auto cap = juce::Rectangle<float> (2.0f * capRadius, 2.0f * capRadius).withCentre (centre);
    g.setColour (palette::black);
    g.fillEllipse (cap.expanded (radius * 0.025f));
    g.setGradientFill ({ palette::bevel, centre.x, cap.getY(), palette::black, centre.x, cap.getBottom(), false });
    g.fillEllipse (cap);
    drawing::spunDisc (g, centre, capRadius * 0.955f, palette::capDark, palette::capLight);

    const auto width = juce::jmax (2.0f, radius * 0.06f);
    juce::Path pointer;
    pointer.startNewSubPath (centre.getPointOnCircumference (radius * 0.38f, angle));
    pointer.lineTo (centre.getPointOnCircumference (radius * 0.94f, angle));
    const auto rounded = [] (float w) { return juce::PathStrokeType (w, juce::PathStrokeType::curved, juce::PathStrokeType::rounded); };
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.strokePath (pointer, rounded (width + 1.4f));
    g.setColour (palette::pointer);
    g.strokePath (pointer, rounded (width));
}

Knob::Knob (juce::AudioProcessorValueTreeState& state, const char* parameterId,
            const juce::StringArray& scaleLabels, float diameter)
    : caption (state.getParameter (parameterId)->getName (64)),
      labels (scaleLabels),
      dialDiameter (diameter),
      attachment (state, parameterId, dial)
{
    dial.setTitle (caption);
    dial.setTextValueSuffix ((" " + state.getParameter (parameterId)->getLabel()).trimEnd());
    addAndMakeVisible (dial);
}

void Knob::resized()
{
    const auto area = getLocalBounds().toFloat().withTrimmedBottom (kCaptionHeight);
    dial.setBounds (juce::Rectangle<float> (dialDiameter, dialDiameter).withCentre (area.getCentre()).toNearestInt());
}

void Knob::parentHierarchyChanged()
{
    // The value pop-up is clipped to the component it lives in, and the knob itself is too small for it.
    dial.setPopupDisplayEnabled (true, true, getParentComponent());
}

void Knob::paint (juce::Graphics& g)
{
    const auto centre = dial.getBounds().toFloat().getCentre();
    const auto radius = dialDiameter * 0.5f;
    const auto labelHeight = radius > 40.0f ? 11.5f : 10.0f;

    // The knob's shadow: a dark one where it meets the panel, and a wide one thrown downwards.
    const auto body = radius - kDialInset;
    drawing::softShadow (g, centre.translated (0.0f, body * 0.10f), body * 0.92f, body * 0.38f, 0.35f);
    drawing::softShadow (g, centre.translated (0.0f, body * 0.04f), body * 0.97f, body * 0.10f, 0.55f);

    for (int i = 0; i < labels.size(); ++i)
    {
        const auto a = angleAt (static_cast<float> (i) / static_cast<float> (labels.size() - 1));
        g.setColour (palette::print);
        g.drawLine ({ centre.getPointOnCircumference (radius, a), centre.getPointOnCircumference (radius + 5.0f, a) }, 1.3f);

        g.setFont (palette::font (labelHeight));
        drawing::printedText (g, labels[i], juce::Rectangle<float> (30.0f, 14.0f).withCentre (centre.getPointOnCircumference (radius + 12.0f + 2.5f * static_cast<float> (labels[i].length()), a)),
                              juce::Justification::centred);
    }

    g.setFont (palette::font (13.0f));
    drawing::printedText (g, caption.toUpperCase(), getLocalBounds().toFloat().removeFromBottom (kCaptionHeight), juce::Justification::centred);
}
